#!/usr/bin/env node
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { readFile, writeFile } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { bootstrapInterval } from "./bench_vjblog_rust_cpp_cached_sqlite_statement_r44.mjs";

const names = ["cpp-component", "rust-interpreter", "rust-cranelift"];
const fields = {
  throughput: "throughputRequestsPerSecond",
  startup: "startupMs",
  p95: "p95Ms",
  cpuPerResponse: "cpuMsPerResponse",
  peakRss: "peakRssBytes",
};
const baselines = {
  "rust-interpreter": { throughput: 0.6345, startup: 0.8862, p95: 2.2579, cpuPerResponse: 8.6386, peakRss: 0.4180 },
  "rust-cranelift": { throughput: 0.7095, startup: 21.9592, p95: 2.1427, cpuPerResponse: 7.1797, peakRss: 0.8878 },
};
const sha256 = value => createHash("sha256").update(value).digest("hex");
const readJson = async path => JSON.parse(await readFile(path, "utf8"));

function screen(candidate, metrics) {
  const median = Object.fromEntries(Object.entries(metrics).map(([key, value]) => [key, value.median]));
  const baseline = baselines[candidate];
  const checks = {
    throughput: median.throughput >= baseline.throughput * 0.95,
    startup: median.startup <= baseline.startup * 1.05,
    p95: median.p95 <= baseline.p95 * 0.95,
    cpuPerResponse: median.cpuPerResponse <= baseline.cpuPerResponse * 0.95,
    peakRss: median.peakRss <= baseline.peakRss * 1.05,
  };
  return {
    decision: Object.values(checks).every(Boolean) ? "screen-pass" : "screen-stop",
    r42BaselineMedians: baseline,
    r44Medians: median,
    checks,
  };
}

async function main() {
  assert.equal(process.argv.length, 3, "Usage: node summarize_vjblog_rust_cpp_cached_sqlite_statement_r44.mjs <acquisition-dir>");
  const acquisition = resolve(process.argv[2]);
  const pairs = [];
  for (let index = 1; index <= 3; index++) {
    const path = join(acquisition, `pair-${String(index).padStart(2, "0")}.json`);
    const pair = await readJson(path);
    assert.equal(pair.pair, index);
    for (const name of names) {
      const run = pair.runs[name];
      assert.ok(run && !run.failure && run.invocation?.exitCode === 0, `${path}: ${name} completed`);
      assert.ok(run.measured && Object.values(run.measured).every(value => Number.isFinite(value) && value > 0));
      const report = await readJson(run.collectorReport);
      const result = report.results?.[0];
      assert.equal(report.results?.length, 1);
      assert.equal(result.warmupRequests, 4096);
      assert.equal(result.validatedResponseBodies, 4096);
      assert.equal(result.validatedResponseHeaders, 4096);
      assert.equal(result.equivalenceValidated, true);
      assert.equal(result.shutdown.forced, false);
      assert.equal(result.shutdown.exitCode, 0);
      assert.deepEqual(result.fixture.beforeShutdown, result.fixture.afterShutdown);
      assert.equal(run.responseReplay.validatedResponses, 4096);
    }
    pairs.push(pair);
  }

  const metrics = {};
  const screening = {};
  for (const candidate of names.slice(1)) {
    metrics[candidate] = Object.fromEntries(Object.entries(fields).map(([metric, field]) => [metric,
      bootstrapInterval(pairs.map(pair => pair.runs[candidate].measured[field] /
        pair.runs["cpp-component"].measured[field]))]));
    screening[candidate] = screen(candidate, metrics[candidate]);
  }

  const scriptPath = fileURLToPath(import.meta.url);
  const scriptHash = sha256(await readFile(scriptPath));
  const sourceManifest = await readJson(join(acquisition, "source-manifest.json"));
  const environment = await readJson(join(acquisition, "environment.json"));
  const executedRunner = sourceManifest.files.find(file =>
    file.path === "scripts/benchmarks/bench_vjblog_rust_cpp_cached_sqlite_statement_r44.mjs");
  assert.ok(executedRunner, "Original source manifest records the runner used for acquisition");
  const summary = {
    schema: "vj.vjblog-rust-cpp-parity-summary/v1",
    status: "acquired-postprocessed",
    target: "aarch64-apple-darwin",
    producers: environment.candidates.map(({ name, binary, buildInfo, binarySha256 }) => ({
      name, binary, buildInfo, binarySha256,
    })),
    workload: {
      profile: "public-read", requests: 4096, warmupRequests: 4096, concurrency: 16,
      pairsPlanned: 3, pairsComplete: 3,
    },
    correctness: {
      allRunsExitZero: true,
      allBodiesValidated: 4096,
      allHeadersValidated: 4096,
      allResponsesReplayed: true,
      allDatabasesUnchanged: true,
      allGracefulShutdown: true,
    },
    postprocessing: {
      reason: "The acquisition runner wrote all three complete pairs, then failed during summary serialization because it referenced an undefined decisions variable. This summary validates and aggregates the retained runs; it reruns no producer.",
      script: "scripts/benchmarks/summarize_vjblog_rust_cpp_cached_sqlite_statement_r44.mjs",
      scriptSha256: scriptHash,
      originalRunnerSha256: executedRunner.sha256,
    },
    statistics: {
      unit: "paired candidate/C++ ratios",
      bootstrapResamples: 10000,
      seed: 20261126,
      interval: "percentile 95%, nearest-rank endpoints at 2.5% and 97.5%, bootstrap median; n=3 screening only",
    },
    metrics,
    screening,
    pairs: pairs.map(pair => ({
      pair: pair.pair,
      order: pair.order,
      runs: Object.fromEntries(Object.entries(pair.runs).map(([name, run]) => [name, {
        measurements: run.measured,
        collectorReport: run.collectorReport,
        responseReplay: run.responseReplay,
      }])),
    })),
  };
  await writeFile(join(acquisition, "summary.json"), `${JSON.stringify(summary, null, 2)}\n`);
  console.log(JSON.stringify({ screening }, null, 2));
}

main().catch(error => {
  console.error(error.stack ?? error);
  process.exitCode = 1;
});
