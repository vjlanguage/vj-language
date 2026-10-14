import assert from "node:assert/strict";
import { createWriteStream, writeFileSync, renameSync } from "node:fs";
import { once } from "node:events";
import http from "node:http";
import { pipeline } from "node:stream/promises";
import { createGzip } from "node:zlib";
import { monitorEventLoopDelay } from "node:perf_hooks";
import { join } from "node:path";
import { prepareProcessResourceObserver, readProcessResourceSnapshot, validateProcessResourceSequence } from "./process_metrics.mjs";
import { telemetryBatch, telemetryExpected, validateTelemetryResponse } from "./telemetry_contract.mjs";

const [output, portText, pidText, observer, durationText, concurrencyText] = process.argv.slice(2);
const port = Number(portText), pid = Number(pidText), durationMs = Number(durationText), concurrency = Number(concurrencyText);
assert.ok(Number.isInteger(port) && port > 0 && port <= 65535);
assert.ok(Number.isInteger(pid) && pid > 0);
assert.ok(Number.isInteger(durationMs) && durationMs >= 1000 && durationMs <= 120000);
assert.ok(Number.isInteger(concurrency) && concurrency > 0 && concurrency <= 128);
assert.deepStrictEqual(process.execArgv, []);
const now = () => process.hrtime.bigint();
const elapsed = begin => Number(now() - begin) / 1e6;
const agent = new http.Agent({ keepAlive: true, maxSockets: concurrency });
let cancelled = false;
for (const signal of ["SIGINT", "SIGTERM"]) process.on(signal, () => { cancelled = true; agent.destroy(); });
const records = createGzip({ level: 1, highWaterMark: 8 * 1024 * 1024 });
const rawPath = join(output, "responses.jsonl.gz.partial");
const stored = createWriteStream(rawPath, { flags: "wx" });
let storageFailure = null;
const storage = pipeline(records, stored).catch(error => { storageFailure = error; cancelled = true; agent.destroy(); });
const budgetBytes = 128 * 1024 * 1024;
stored.on("drain", () => {
  if (stored.bytesWritten > budgetBytes) {
    storageFailure ??= new Error("Compressed response storage budget exceeded");
    cancelled = true; agent.destroy();
  }
});
let backpressureMs = 0, validationMs = 0, next = 0, reused = 0;
let batch = [], batchBytes = 0;
const latencies = [];
const loopDelay = monitorEventLoopDelay({ resolution: 10 });
const report = { schema: "vj-telemetry-sustained-client/v1", performanceAcceptance: false,
  durationMs, concurrency, failure: null, processResources: {}, observerAdmission: prepareProcessResourceObserver(observer),
  loadContract: "POST /v1/aggregate; 32 fixed events; sequential fixed-width batch ID; every response independently validated",
  storageBudgetBytes: budgetBytes };

function request(index) {
  const batchId = `load_${String(index).padStart(10, "0")}`;
  const body = telemetryBatch(batchId);
  return new Promise((resolve, reject) => {
    const start = now();
    let received = null, incoming = null, timer;
    const chunks = [];
    let size = 0, settled = false;
    const finish = error => {
      if (settled) return;
      settled = true; clearTimeout(timer);
      const row = { index, batchId, latencyNs: Number(now() - start), reusedSocket: outgoing.reusedSocket,
        response: received ?? (incoming ? { statusCode: incoming.statusCode, rawHeaders: incoming.rawHeaders,
          partialBodyBase64: Buffer.concat(chunks).toString("base64") } : null), failure: error?.message ?? null };
      if (error) { error.record = row; reject(error); } else resolve(row);
    };
    const outgoing = http.request({ hostname: "127.0.0.1", port, path: "/v1/aggregate", method: "POST", agent,
      headers: { "content-type": "application/json; charset=utf-8", "content-length": Buffer.byteLength(body) } }, response => {
      incoming = response;
      response.on("data", chunk => {
        size += chunk.length;
        if (size > 1024 * 1024) { outgoing.destroy(new Error("Response storage limit exceeded")); return; }
        chunks.push(chunk);
      });
      response.once("end", () => {
        received = { statusCode: response.statusCode, rawHeaders: response.rawHeaders,
          body: Buffer.concat(chunks).toString("utf8") };
        finish();
      });
      response.once("error", finish);
      response.once("aborted", () => finish(new Error("Response aborted")));
      response.once("close", () => { if (!response.complete) finish(new Error("Incomplete response")); });
    });
    timer = setTimeout(() => outgoing.destroy(new Error("Absolute request deadline exceeded")), 10000);
    outgoing.once("error", finish);
    outgoing.end(body);
  });
}

async function retain(row) {
  if (storageFailure) throw storageFailure;
  if (stored.bytesWritten > budgetBytes) throw new Error("Compressed response storage budget exceeded");
  const line = JSON.stringify(row) + "\n";
  batch.push(line); batchBytes += Buffer.byteLength(line);
  if (batchBytes >= 256 * 1024) await flushBatch();
}

async function flushBatch() {
  if (batchBytes === 0) return;
  const encoded = batch.join("");
  batch = []; batchBytes = 0;
  const start = now();
  if (!records.write(encoded)) {
    await once(records, "drain");
    backpressureMs += elapsed(start);
  }
}

try {
  const resourcesStart = readProcessResourceSnapshot(pid, observer);
  report.processResources.start = resourcesStart;
  const clientCpuStart = process.cpuUsage();
  const began = now();
  loopDelay.enable();
  let failure = null;
  await Promise.all(Array.from({ length: concurrency }, async () => {
    try {
      while (!failure && !cancelled && elapsed(began) < durationMs) {
        const row = await request(next++);
        try {
          const validationStart = now();
          validateTelemetryResponse(row.response, telemetryExpected(row.batchId));
          validationMs += elapsed(validationStart);
        } catch (error) { error.record = row; throw error; }
        await retain(row);
        latencies.push(row.latencyNs);
        if (row.reusedSocket) reused++;
      }
    } catch (error) {
      failure ??= error;
      if (error.record) {
        error.record.failure = error.message;
        writeFileSync(join(output, `failure-${error.record.index}.json`), JSON.stringify(error.record));
      }
    }
  }));
  report.loadDurationMs = elapsed(began);
  const clientCpu = process.cpuUsage(clientCpuStart);
  loopDelay.disable();
  const resourcesEnd = readProcessResourceSnapshot(pid, observer);
  report.processResources.end = resourcesEnd;
  validateProcessResourceSequence([resourcesStart, resourcesEnd]);
  if (failure) throw failure;
  if (cancelled) throw new Error("Acquisition cancelled");
  assert.equal(next, latencies.length);
  assert.ok(latencies.length > 0);
  latencies.sort((a, b) => a - b);
  Object.assign(report, { validResponses: latencies.length, reusedSockets: reused,
    latencyP95Ms: latencies[Math.ceil(latencies.length * .95) - 1] / 1e6,
    throughput: latencies.length / (report.loadDurationMs / 1000),
    cpuMsPerValidResponse: (resourcesEnd.cpuTotalMs - resourcesStart.cpuTotalMs) / latencies.length,
    peakRssBytesThroughLoad: resourcesEnd.peakResidentSetBytes,
    clientCpuMs: (clientCpu.user + clientCpu.system) / 1000,
    clientCpuFractionOfOneCore: (clientCpu.user + clientCpu.system) / 1000 / report.loadDurationMs,
    eventLoopDelayMeanMs: loopDelay.mean / 1e6, eventLoopDelayMaxMs: loopDelay.max / 1e6,
    responseValidationMs: validationMs, storageBackpressureMs: backpressureMs });
} catch (error) {
  report.failure = error.stack;
  process.exitCode = 1;
} finally {
  agent.destroy(); loopDelay.disable();
  try { await flushBatch(); } catch (error) { storageFailure ??= error; }
  records.end(); await storage;
  if (stored.bytesWritten > budgetBytes) storageFailure ??= new Error("Final compressed response storage budget exceeded");
  if (storageFailure) { report.failure ??= storageFailure.stack; process.exitCode = 1; }
  if (!storageFailure) renameSync(rawPath, join(output, "responses.jsonl.gz"));
  report.compressedResponseBytes = stored.bytesWritten;
  report.capacityEvidenceQualified = !report.failure && report.storageBackpressureMs === 0 && report.clientCpuFractionOfOneCore < .6;
  const reportPath = join(output, "client-summary.json");
  writeFileSync(reportPath, JSON.stringify(report, null, 2) + "\n", { flag: "wx" });
}
