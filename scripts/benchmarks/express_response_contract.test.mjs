import assert from "node:assert/strict";
import test from "node:test";
import http from "node:http";
import { once } from "node:events";
import { qualifiedHealth, validateJsonResponse, encodeResponseEvidence, decodeResponseEvidence, ResponseContractError, requestOnce, cpuPerValidatedResponse } from "./express_response_contract.mjs";

const health = { statusCode: 200, body: '{"status":"ok"}', headers: { "content-type": "application/json; charset=utf-8" } };

test("health requires exact complete JSON, status and required header", () => {
  assert.equal(qualifiedHealth(health), true);
  assert.equal(qualifiedHealth({ ...health, statusCode: 503 }), false);
  for (const body of ['prefix {"status":"ok"}', '{"status":"ok"} suffix', '{"status":"ok","unexpected":true}', '{"status":"ok"']) {
    assert.throws(() => qualifiedHealth({ ...health, body }), ResponseContractError);
  }
  for (const contentType of ["", "text/plain", "application/jsonp"]) {
    assert.throws(() => qualifiedHealth({ ...health, headers: { "content-type": contentType } }));
  }
});

test("load responses have the same exact validation contract", () => {
  assert.doesNotThrow(() => validateJsonResponse(health, health.body, "load"));
  assert.throws(() => validateJsonResponse({ ...health, statusCode: 201 }, health.body, "load"));
  assert.throws(() => validateJsonResponse({ ...health, body: "{}" }, health.body, "load"));
});

test("compressed evidence preserves response bytes and unsorted timing samples", async () => {
  const record = { schema: "vj-express-response-evidence/v1", samples: [
    { index: 1, latencyMs: 0.125, body: "line one\nquoted \"body\" \\ 中文" },
    { index: 0, latencyMs: 9.5, body: health.body },
  ] };
  const encoded = await encodeResponseEvidence(record);
  assert.deepEqual(await decodeResponseEvidence(encoded), record);
  await assert.rejects(() => decodeResponseEvidence(encoded.subarray(0, encoded.length - 5)));
});

test("unavailable CPU stays unknown", () => {
  assert.equal(cpuPerValidatedResponse(null, 4032), null);
  assert.equal(cpuPerValidatedResponse(Number.NaN, 4032), null);
  assert.equal(cpuPerValidatedResponse(1, 0), null);
  assert.equal(cpuPerValidatedResponse(100, 400), 0.25);
});

test("truncated HTTP responses reject instead of leaving a pending request", { timeout: 2000 }, async () => {
  const server = http.createServer((_request, response) => {
    response.writeHead(200, { "content-length": "100", "content-type": "application/json" });
    response.flushHeaders();
    response.write("short");
    setTimeout(() => response.destroy(), 25);
  });
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  try {
    await assert.rejects(requestOnce(server.address().port, "/", { timeoutMs: 1000 }), /aborted|closed|reset|hang up/i);
  } finally {
    server.closeAllConnections();
    await new Promise(resolve => server.close(resolve));
  }
});

test("an absolute request deadline bounds a continuously trickling response", { timeout: 2000 }, async () => {
  let interval;
  const server = http.createServer((_request, response) => {
    response.writeHead(200);
    response.flushHeaders();
    interval = setInterval(() => response.write("x"), 10);
  });
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  try {
    await assert.rejects(requestOnce(server.address().port, "/", { timeoutMs: 80 }), /deadline/);
  } finally {
    clearInterval(interval);
    server.closeAllConnections();
    await new Promise(resolve => server.close(resolve));
  }
});
